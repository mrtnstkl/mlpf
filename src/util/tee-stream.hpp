#include <iostream>
#include <streambuf>

class tee_streambuf : public std::streambuf
{
public:
	tee_streambuf(std::streambuf *a, std::streambuf *b) : a_(a), b_(b) {}
	void set_first(std::streambuf *a) noexcept { a_ = a; }

	void set_second(std::streambuf *b) noexcept { b_ = b; }

protected:
	int_type overflow(int_type ch) override
	{
		if (traits_type::eq_int_type(ch, traits_type::eof()))
			return traits_type::not_eof(ch);

		const auto c = traits_type::to_char_type(ch);

		const auto r1 = a_->sputc(c);
		const auto r2 = b_->sputc(c);

		if (traits_type::eq_int_type(r1, traits_type::eof()) || traits_type::eq_int_type(r2, traits_type::eof()))
			return traits_type::eof();

		return ch;
	}

	std::streamsize xsputn(const char *s, std::streamsize n) override
	{
		const auto n1 = a_->sputn(s, n);
		const auto n2 = b_->sputn(s, n);

		return n1 < n2 ? n1 : n2;
	}

	int sync() override
	{
		const auto r1 = a_->pubsync();
		const auto r2 = b_->pubsync();

		return (r1 == 0 && r2 == 0) ? 0 : -1;
	}

private:
	std::streambuf *a_;
	std::streambuf *b_;
};

class tee_ostream : public std::ostream
{
public:
	tee_ostream(std::ostream &a, std::ostream &b) : std::ostream(nullptr), buf_(a.rdbuf(), b.rdbuf()) { rdbuf(&buf_); }

	void set_first(std::ostream &a)
	{
		flush();
		buf_.set_first(a.rdbuf());
	}

	void set_second(std::ostream &b)
	{
		flush();
		buf_.set_second(b.rdbuf());
	}

	void set_destinations(std::ostream &a, std::ostream &b)
	{
		flush();
		buf_.set_first(a.rdbuf());
		buf_.set_second(b.rdbuf());
	}

	tee_ostream(const tee_ostream &) = delete;
	tee_ostream &operator=(const tee_ostream &) = delete;
	tee_ostream(tee_ostream &&) = delete;
	tee_ostream &operator=(tee_ostream &&) = delete;

private:
	tee_streambuf buf_;
};

class null_streambuf : public std::streambuf
{
protected:
	int_type overflow(int_type ch) override { return traits_type::not_eof(ch); }

	std::streamsize xsputn(const char *, std::streamsize n) override { return n; }
};
