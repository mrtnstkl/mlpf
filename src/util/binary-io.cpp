#include "binary-io.h"

#include <ios>
#include <string>

binary_writer::binary_writer(const char* file, bool append)
{
	file_.open(file, std::ios::out | std::ios::binary | (append ? std::ios::app : std::ios_base::openmode(NULL)));
}

binary_writer::~binary_writer()
{
	file_.close();
}

binary_writer::binary_writer(binary_writer&& other) noexcept: file_(std::move(other.file_))
{
}

binary_writer& binary_writer::operator=(binary_writer&& other) noexcept
{
	if (this == &other)
		return *this;
	file_ = std::move(other.file_);
	return *this;
}

bool binary_writer::good() const
{
	return file_.good();
}

void binary_writer::write(const void* data, size_t size)
{
	file_.write((const char *)data, size);
}

void binary_writer::write(char byte, size_t amount)
{
	for (size_t i = 0; i < amount; ++i)
	{
		file_.put(byte);
	}
}

void binary_writer::seek(size_t position)
{
	file_.seekp(position);
}

size_t binary_writer::head_position()
{
	return file_.tellp();
}

void binary_writer::close()
{
	file_.close();
}


binary_reader::binary_reader(const char* file)
	: path_(file)
{
	open();
}

binary_reader::~binary_reader()
{
	file_.close();
}

binary_reader::binary_reader(binary_reader&& other) noexcept: file_(std::move(other.file_))
{
}

binary_reader& binary_reader::operator=(binary_reader&& other) noexcept
{
	if (this == &other)
		return *this;
	file_ = std::move(other.file_);
	return *this;
}

bool binary_reader::open()
{
	file_.open(path_, std::ios::in | std::ios::binary);
	return good();
}

void binary_reader::read(void* destination, size_t amount)
{
	file_.read((char*)destination, amount);
}

std::string binary_reader::get_line(char delimiter)
{
	std::string str;
	if (!std::getline(file_, str, delimiter))
		str = ""; // eof case
	return str;
}

void binary_reader::get_line(std::string& destination, char delimiter)
{
	std::getline(file_, destination, delimiter);
}

void binary_reader::seek(int64_t position)
{
	file_.seekg(position);
}

uint64_t binary_reader::file_size()
{
	const auto temp = file_.tellg();
	file_.seekg(0, std::ifstream::end);
	const auto len = file_.tellg();
	file_.seekg(temp);
	return len;
}

uint64_t binary_reader::head_position()
{
	return file_.tellg();
}

void binary_reader::close()
{
	file_.close();
}

